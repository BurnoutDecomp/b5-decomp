#include "SDKs/EATech/include/Apt/AptLinker.h"

#include <cstring>   // strcpy

#include "SDKs/EATech/include/Apt/AptFile.h"
#include "SDKs/EATech/include/Apt/AptLoader.h"
#include "SDKs/EATech/include/Apt/AptTarget.h"               // gpAptTarget, mpLoader, mpAnimationTarget, mpLinker
#include "SDKs/EATech/include/Apt/AptAnimationTarget.h"      // GetRootDisplayList
#include "SDKs/EATech/include/Apt/AptDisplayList.h"          // removeObject, AsState
#include "SDKs/EATech/include/Apt/AptDisplayListState.h"     // insert
#include "SDKs/EATech/include/Apt/AptCIH.h"                  // AptCIH ctor/new, ReplaceZombieChild, ClearCIH, SetDirtyState, ForceCleanNativeHash
#include "SDKs/EATech/include/Apt/AptCharacterInst.h"        // AptCharacterInst, GetRenderItemWritable
#include "SDKs/EATech/include/Apt/AptCharacterLevelInst.h"   // the level instance AptLinker::Update builds (vtable 0x82145FD0)
#include "SDKs/EATech/include/Apt/AptCharacterSpriteInstBase.h" // mnGotoFrame / mnClipActionFlags (the linked anim inst's sprite-base)
#include "SDKs/EATech/include/Apt/AptCharacterAnimationInst.h"
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"       // setIsDefined, setGCRoot
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"    // getVariable
#include "SDKs/EATech/include/Apt/AptCharacterHelper.h"      // _AptGetAnimationAtLevel
#include "SDKs/EATech/include/Apt/AptSavedInputCheckpoints.h"// gpAptSavedInputCheckpoints, CanLinkPendingFiles, AllLinked
#include "SDKs/EATech/include/Apt/StringAsVectorPolicy.h"    // pending-file heap storage
#include "SDKs/EATech/include/Apt/AptScriptFunctionBase.h"   // GetParentAnim (the ReplaceReferences owner tests)
#include "SDKs/EATech/include/Apt/AptNativeHash.h"           // gpAptClassRegistry->RegisterReferences
#include "SDKs/EATech/Apt/AptValueGCPoolManager.h"           // AptValueGC_PoolManager (the live-value walk)
#include "SDKs/EATech/include/Apt/AptDefine.h"               // gpGCPoolManager (off_8324D834)
#include "SDKs/EATech/include/Apt/AptString/EAString.h"
#include "SDKs/EATech/include/Apt/Apt.h"                      // AptUserFunctions -- the gAptFuncs link-notify slots
#include "eathread/eathread_storage.h"                        // EA::Thread::ThreadLocalStorage (gAptTargetTls)

// =====================================================================
//  Sibling-owned callees/globals referenced below; declared here so this TU
//  links against their single homes (noted per symbol).
// =====================================================================

// The shared Apt action interpreter instance (X360 &dword_8324E760). Defined in
// AptGlobals.cpp.
extern AptActionInterpreter gAptActionInterpreter;            // &dword_8324E760

// @0x82AE4DF0 / PS3 _Z17ReplaceReferencesP8AptValueS0_PS0_i --
// ReplaceReferences(pOld, pNew, ppTable, nCount): retarget every live reference
// from pOld to pNew across the value graph. HOMED at the bottom of this TU (with
// the ReferenceReplaceCb / AptRegisterGlobalReferences machinery it drives).
void ReplaceReferences(AptValue* pOld, AptValue* pNew, AptValue** ppTable, int nCount);

// AptAnimationTarget::RunActions @0x82B0C9B0 -- flush the queued deferred ActionScript
// actions for the director; now called directly on the member (the AptAnimationTarget_RunActions shim is retired).

// The saved-input playback stream base -- non-null while a recorded session replays
// (gates Update's checkpoint logic). Defined in AptGlobals.cpp (null = replay off,
// the shipped default).
extern const unsigned char* gpAptSavedInputStream;

// The host user-function table (X360 dword_8324E818). Defined once in CgsAptAux.cpp.
extern AptUserFunctions gAptFuncs;                             // dword_8324E818

// The saved-input recorder's two globals: dword_8324E518 is "recording enabled" (0 at the shipped default),
// dword_8324D820 is the frame tag stamped into each record.
extern int      gAptInputRecorderEnabled;                      // dword_8324E518
extern uint32_t gAptInputRecorderTag;                          // dword_8324D820

unsigned int AptGetSwfVersion();
void AptSetSwfVersion(int nVersion);

// ---------------------------------------------------------------------
// AptLinker::AptLinker -- inline body emitted inside AptTarget::AptTarget
// @0x82B00160 (head=null; mPendingFiles is an empty SBO vector pointing at its
// own inline buffer). Reproduced here as the standalone ctor.
// ---------------------------------------------------------------------
AptLinker::AptLinker()
{
}

// ---------------------------------------------------------------------
// AptLinker::Notify -- @0x82B00938.
//   Scan mPendingFiles for an entry whose pData == pFile->pData. If found, just
//   drop the incoming ref (it is already pending). If not found, push_back it
//   (sub_82B00498 == vector<AptFilePtr>::Insert at end), which takes the ref.
//   The owning parameter releases its reference on either exit.
// ---------------------------------------------------------------------
void AptLinker::Notify(AptFilePtr file)
{
    PendingFileVector::DbgIterator it = mPendingFiles.Begin();
    const PendingFileVector::DbgIterator itEnd = mPendingFiles.End();
    for (; it != itEnd; ++it)
    {
        if (it->Get() == file.Get())
            return;
    }

    mPendingFiles.PushBack(file);
}

// ---------------------------------------------------------------------
// GlobalNotificationFunction -- @0x82B00C78 (the loader's "file linked" hop).
//   AptLoader::notify hands every just-linked AptFile here; the function takes a
//   local reference, resolves the CURRENT target off the Apt target TLS
//   (unk_8324E814 -> value+0x20 == mpLinker), and forwards the handle into that
//   target's linker pending list. During saved-input replay, the loader
//   notification also marks the named checkpoint ready for the next phase.
// ---------------------------------------------------------------------
extern EA::Thread::ThreadLocalStorage gAptTargetTls;   // unk_8324E814

void GlobalNotificationFunction(AptFilePtr file)
{
    static_cast<AptTarget*>(gAptTargetTls.GetValue())->mpLinker->Notify(file);

    if (gpAptSavedInputStream)
    {
        AptSavedInputCheckpoints::updateState(*gpAptSavedInputCheckpoints, file.pData->mFileName,
                                              E_APT_SAVED_INPUT_PENDING, E_APT_SAVED_INPUT_LINKED,
                                              E_APT_SAVED_INPUT_LOADED);
    }
}

// ---------------------------------------------------------------------
// AptLinker::CancelLoad -- @0x82AFAE18.
//   Drop the record of the file being linked into pCIH, if there is one.
// ---------------------------------------------------------------------
void AptLinker::CancelLoad(AptCIH* pCIH)
{
    ThingyList::Iterator it = FindThingy(pCIH);

    if (it != mThingies.End())
        mThingies.Erase(it);
}

// ---------------------------------------------------------------------
// AptLinker::ConvertToZombie -- @0x82B00A18.
//   A node whose file is not linked yet (state 1) becomes a zombie: its file is marked, a new empty node takes its
//   place in the parent or in the root display list, and every reference moves to the new node. Any other node is
//   only marked as waiting for its file (state 3) and returned unchanged.
// ---------------------------------------------------------------------
AptCIH* AptLinker::ConvertToZombie(AptCIH* pCIH)
{
    if (pCIH->GetCIHState() == 1)
    {
        ThingyList::Iterator it = FindThingy(pCIH);
        AptLinkerThingyPtr pThingy(*it);
        AptFile* pFile = pThingy->GetFile().Get();
        if (pFile->mnState != AptFile::Zombie)
        {
            mThingies.Erase(it);
            pFile->setState(AptFile::Zombie);
        }

        AptCIH* pNew = new AptCIH(0, pCIH->GetDisplayListParent());
        if (pCIH->mpDisplayListParent)
        {
            pCIH->GetDisplayListParent()->ReplaceZombieChild(pNew, pCIH);
            pCIH->AddRef();
            pCIH->setIsDefined(true);
        }
        else
        {
            pNew->GetCharacterInst()->CopyRenderDataFrom(pCIH->GetCharacterInst());
            pNew->GetCharacterInst()->SetDepth(pCIH->GetDepth());

            AptCIH* pPrevious = pCIH->GetDisplayListPrevious();
            GetTargetSim()->mpAnimationTarget->GetRootDisplayList()->removeObject(pCIH);
            pCIH->AddRef();
            pCIH->setIsDefined(true);
            GetTargetSim()->mpAnimationTarget->GetRootDisplayList()->AsState()->insert(pPrevious, pNew);
        }

        pNew->AddRef();
        pCIH->setGCRoot(1);
        ReplaceReferences(pCIH, pNew, 0, 0);
        return pNew;
    }
    else
    {
        pCIH->SetCIHState(3);
        return pCIH;
    }
}

// ---------------------------------------------------------------------
// AptLinker::Load -- @0x82B06660.
//   loadMovie / unloadMovie: resolve the target node, find or request the file, and record the pair for Update. An
//   empty name unloads: the node gets a file that is already in the unloaded state.
// ---------------------------------------------------------------------
void AptLinker::Load(EAStringC* pName, EAStringC lFileName)
{
    AptValue* pVar = gAptActionInterpreter.getVariable(_AptGetAnimationAtLevel(0), 0, &lFileName,
                                                       1, 1, 0);   // ARTIST 0x82B06694..0x82B066A0: r7 = 1, r8 = 1, r9 = 0
    if (pVar && pVar->isCIH())
    {
        AptCIH* pCIH = static_cast<AptCIH*>(pVar);
        AptFilePtr pFile;

        const bool bUnload = (*pName == EAStringC(""));
        if (!bUnload)
        {
            pFile = GetTargetSim()->mpLoader->IsLoaded(*pName);
            if (!pFile)
            {
                pFile = GetTargetSim()->mpLoader->Load(*pName);
                if (pFile->mnState == AptFile::Unloaded)
                {
                    pFile->setState(static_cast<AptFile::State>(pFile->mnField12));
                    if (pFile->mnState == AptFile::Resolved)
                        Notify(pFile);
                }
            }
            else
            {
                Notify(pFile);
            }
        }

        pCIH->setIsDefined(true);
        pCIH->SetCIHState(3);
        pCIH->SetDirtyState(false, false);

        // A new load replaces the one still pending for this node.
        ThingyList::Iterator it = FindThingy(pCIH);
        if (it != mThingies.End())
            mThingies.Erase(it);

        if (pFile.Get())
        {
            mThingies.PushFront(new AptLinkerThingy(pFile, pCIH));
        }
        else if (!pCIH->GetCharacterInst()->IsLevelInst())
        {
            if (!pCIH->IsAnimationInst())
            {
                AptFilePtr pUnloaded(new AptFile(*pName));
                pFile = pUnloaded;
                pFile->setState(AptFile::Unloaded);
                mThingies.PushFront(new AptLinkerThingy(pFile, pCIH));
            }
            else
            {
                AptFilePtr pUnloaded(new AptFile(*pName));
                pUnloaded->setState(AptFile::Unloaded);
                mThingies.PushFront(new AptLinkerThingy(pUnloaded, pCIH));
            }
        }
    }
}

// ---------------------------------------------------------------------
// AptLinker::Update -- @0x82B0CC68.
//   Tick the loader. Unload the nodes whose file is in the unloaded state: they become zombies or get an empty level
//   instance. Then give every node waiting for a pending file its animation instance, tell the host, and at the end
//   empty the pending list and run the actions the new movies queued.
// ---------------------------------------------------------------------
void AptLinker::Update()
{
    GetTargetSim()->mpLoader->Update();

    if (gpAptSavedInputStream &&
        !AptSavedInputCheckpoints::CanLinkPendingFiles(*gpAptSavedInputCheckpoints))
        return;

    ThingyList::Iterator it = mThingies.Begin();
    int32_t nPending = mPendingFiles.Size();
    PendingFileVector::DbgIterator itPending = mPendingFiles.Begin();

    for (; it != mThingies.End(); ++it)
    {
        AptLinkerThingyPtr pThingy(*it);

        if (pThingy->GetCIH() != NULL && pThingy->GetFile()->mnState == AptFile::Unloaded)
        {
            AptCIH* pCIH = pThingy->mpCIH;
            const int32_t nDepth = pCIH->GetDepth();
            pCIH->SetCIHState(0);
            pCIH->ClearCIH(false);

            if (pCIH->GetCIHState() == 1)
            {
                ConvertToZombie(pCIH)->GetCharacterInst()->SetDepth(nDepth);
            }
            else
            {
                pCIH->SetCharacterInst(new AptCharacterLevelInst(NULL), true);
                pCIH->GetCharacterInst()->SetDepth(nDepth);
                mThingies.Erase(it);
            }

            it = mThingies.Begin();
            if (it == mThingies.End())
                break;
        }
    }

    while (itPending != mPendingFiles.End())
    {
        bool bRestart = false;
        AptFilePtr pFile(*itPending);

        for (ThingyList::Iterator itFile = mThingies.Begin(); itFile != mThingies.End(); ++itFile)
        {
            AptLinkerThingyPtr pThingy(*itFile);

            if (pThingy->GetFile().Get() == pFile.Get() && !pThingy->mbLinked)
            {
                AptCharacterAnimationInst* pInst =
                    new AptCharacterAnimationInst(static_cast<AptCharacter*>(pFile->mpData), pFile);
                AptCIH* pCIH = pThingy->mpCIH;

                if (static_cast<int>(AptGetSwfVersion()) == 0)
                    AptSetSwfVersion(pInst->GetSwfVersion());

                if (pCIH->GetCharacterInst()->GetNativeHash() != NULL)
                {
                    pCIH->ClearCIH(true);
                    pCIH->ForceCleanNativeHash();
                }

                pCIH->SetCIHState(0);
                pCIH->SetCharacterInst(pInst, true);
                pCIH->setIsDefined(true);
                pCIH->GetSpriteInstBase()->mnGotoFrame = -1;
                pCIH->GetSpriteInstBase()->mbJustLoaded = 1;
                pCIH->SetDirtyState(true, false);
                pCIH->tick();
                pCIH->SetDirtyState(true, true);
                pThingy->mbLinked = true;

                if (gAptFuncs.pfnLoadAnimationCompleted)
                    gAptFuncs.pfnLoadAnimationCompleted(pFile->mFileName.GetBuffer(), pCIH->GetInstanceName().GetBuffer());

                // The saved-input record of a linked file: the tick, tag 6, then the file name; its size is a multiple of 4.
                if (gAptInputRecorderEnabled)
                {
                    struct LinkCheckpointRecord
                    {
                        int32_t mnTick;        // var_1A0  <- dword_8324D820
                        char    mcTag;         // var_19C
                        char    macName[256];  // var_19B
                    } lRecord;

                    int32_t nLength = pFile->mFileName.GetLength();
                    lRecord.mnTick = static_cast<int32_t>(gAptInputRecorderTag);
                    lRecord.mcTag = 6;
                    strcpy(lRecord.macName, pFile->mFileName.GetBuffer());

                    nLength += 6;
                    if ((nLength & 3) != 0)
                        nLength = (nLength + 4) & ~3;

                    gAptFuncs.pfnDebugAddSavedInput(reinterpret_cast<AptSavedInputRecord*>(&lRecord), nLength);
                }

                // The host's callback may have loaded another file: start over on the changed list.
                if (nPending != mPendingFiles.Size())
                {
                    nPending = mPendingFiles.Size();
                    itPending = mPendingFiles.Begin();
                    bRestart = true;
                    break;
                }
            }
        }

        if (!bRestart)
            ++itPending;
    }

    if (gpAptSavedInputStream)
        AptSavedInputCheckpoints::AllLinked(*gpAptSavedInputCheckpoints);

    if (nPending > 0)
    {
        PendingFileVector lLinked;
        mPendingFiles.Swap(lLinked);
        GetTargetSim()->mpAnimationTarget->RunActions();
    }
}

// ---------------------------------------------------------------------
// The SWF version of the running movies (dword_8324E530), 0 until AptLinker::Update links the first file. The
// ActionScript operators test it for 7, whose undefined values compare and convert differently.
// ---------------------------------------------------------------------
int gnAptSwfVersion = 0;   // dword_8324E530

unsigned int AptGetSwfVersion()
{
    return static_cast<unsigned int>(gnAptSwfVersion);
}

void AptSetSwfVersion(int nVersion)
{
    gnAptSwfVersion = nVersion;
}

// ---------------------------------------------------------------------
// AptLinker::isFileImported -- for each thingy the linker tracks, hand its file a
// FRESH COUNTED COPY of the candidate (AptFile::isFileImported consumes its
// argument each probe -- the console's per-iteration lwarx/stwcx IncRef); a hit
// answers true. Either way the ORIGINAL candidate handle is consumed at exit
// (Dispose + null), matching the asm's shared tail.
// ---------------------------------------------------------------------
int AptLinker::isFileImported(AptFilePtr candidate)
{
    for (ThingyList::Iterator it = mThingies.Begin(); it != mThingies.End(); ++it)
    {
        if ((*it)->mpFile->isFileImported(candidate))
            return true;
    }
    return false;
}

// =====================================================================
// ReplaceReferences @0x82AE4DF0 / PS3 _Z17ReplaceReferencesP8AptValueS0_PS0_i
// @0xF219B4 -- retarget every live reference from pOld to pNew across the GC
// value graph, plus the ReferenceReplaceCb / AptRegisterGlobalReferences
// machinery it drives. HOMED here (the same B4 module region as AptGetSwfVersion
// above -- B4 PDB 0x004268b0 sits beside it). Decompiled faithfully from the
// X360 ARTIST.XEX; every layout-bearing access goes through the x64-pinned named
// members/accessors (AptValue bitfield, AptCIH zombie/CIHState fields,
// AptScriptFunctionBase::GetParentAnim).
// =====================================================================

// The staging globals the swapped-in callback consumes (X360 .bss
// dword_8324E554..dword_8324E564; the PS3 external-ELF symbol spellings are kept
// verbatim, including the 'Refernce' typo).
static AptValue* gpRefernceValue        = 0;   // dword_8324E554 (the value being replaced)
static AptValue* gpRefernceValueReplace = 0;   // off_8324E558  (the replacement; null = drop)
static int       pnRefCount             = 0;         // dword_8324E55C (old references still to retarget)
static int       nTemp1                 = 0;         // dword_8324E560 (pool-walk visit counter)
static int       nTemp2                 = 0;         // dword_8324E564 (table-walk visit counter)

// dword_82F7337C -- the "use the snapshot table" mode gate ReplaceReferences
// reads (its only referencer in the ARTIST dump). Rodata VALUE RECOVERED (the
// 0x82F7337C dump): the shipped word is 0x00000001, so snUseNewWay == 1 --
// matching the shipped caller (CleanRemList snapshots + frees the live-value
// table purely to feed this path).
static int snUseNewWay = 1;   // dword_82F7337C (dump-pinned: 0x00000001)

// The GC live-value pool POINTER (off_8324D834) is gpGCPoolManager, declared by
// AptDefine.h (included above) and wired by AptAllocatorInitialize @0x82ADD118.
// UNIFIED 2026-08-11: this walk used to run over the namespace-scope
// `AptValueGC_PoolManager gAptValueGCPool` object -- a second C++ home for the one
// console slot that was permanently EMPTY (its (0,0) ctor takes the DogmaAllocator
// static-init early-out), so the live-value arm below never visited a value. The
// console loads the slot as a pointer and passes it as `this`: ReplaceReferences
// @0x82AE4E24 `lwz r3, off_8324D834@l(r28); bl ...GetFirstAptValue` and @0x82AE4F3C
// for GetNextAptValue -- with no null test (the slot is live between
// AptAllocatorInitialize and AptAllocatorShutdown @0x82AE9298).
//
// The shared sentinels/registry (AptGlobals.cpp / AptObject.cpp).
extern AptCIH*                gpAptEmptyCIH;      // dword_8324D700 (the pinned EmptyCIH)
extern AptValue*              gpUndefinedValue;   // off_8324D814 (the shared undefined)
extern AptNativeHash*         gpAptClassRegistry; // dword_8324E2D4 (AptObject.cpp)

// ---------------------------------------------------------------------
// AptRegisterGlobalReferences @0x82AE38B8 (B4 PDB: `void __cdecl
// AptRegisterGlobalReferences()`) -- run RegisterReferences over the process-
// global holders: every target instance's animation director (the off_8324E570
// list through mpNext == i[9]) and the Object.registerClass registry hash.
// ---------------------------------------------------------------------
void AptRegisterGlobalReferences()
{
    for (AptTarget* lpTarget = gpAptTargetCurrent; lpTarget != 0;
         lpTarget = lpTarget->mpNext)                                   // i = i[9]
    {
        lpTarget->mpAnimationTarget->RegisterReferences();              // (i[6] == +0x18)
    }
    if (gpAptClassRegistry != 0)                                  // dword_8324E2D4
        gpAptClassRegistry->RegisterReferences(0);
}

// ---------------------------------------------------------------------
// ReferenceReplaceCb @0x82AE4B28 -- the reference-registration callback
// ReplaceReferences swaps into AptValue::sReferenceRegistrationCb
// (dword_8324E4E8). Every RegisterReferences pass then routes each held slot
// here: a slot still holding gpRefernceValue is repointed at the replacement (or
// a sentinel) with the refcounts / zombie counts balanced. The callback edits the registered slot in place.
// ---------------------------------------------------------------------
static void ReferenceReplaceCb(const AptValue* pOwner, AptValue*& slot,
                                const char* /*pDebugName*/, int nFlag)
{
    AptValue* const pOld = slot;
    if (pOld == gpRefernceValue && nFlag != 2)
    {
        if (pOld->isCIH(true))
        {
            if (gpRefernceValueReplace == 0)
            {
                if (pOwner && pOwner->isScriptFunction())
                {
                    // ARTIST tests the owner's type once more here (0x82AE4BCC, 0x82AE4C6C).
                    if (pOwner->isScriptFunction())
                    {
                        if (static_cast<const AptScriptFunctionBase*>(pOwner)->GetParentAnim() == pOld)
                            static_cast<AptCIH*>(pOld)->DecZombieCount();
                        slot = gpAptEmptyCIH;
                    }
                }
                else if (nFlag == 1)
                {
                    slot = gpAptEmptyCIH;
                }
                else
                {
                    slot = gpUndefinedValue;
                }
            }
            else
            {
                if (pOwner && pOwner->isScriptFunction())
                {
                    if (pOwner->isScriptFunction())
                    {
                        if (static_cast<const AptScriptFunctionBase*>(pOwner)->GetParentAnim() == pOld
                            && static_cast<AptCIH*>(pOld)->GetCIHState() != 1)
                        {
                            static_cast<AptCIH*>(pOld)->DecZombieCount();
                            slot = !gpRefernceValueReplace->isCIH() ? gpAptEmptyCIH : gpRefernceValueReplace;
                            if (slot == gpRefernceValueReplace)
                                gpRefernceValueReplace->AddRef();
                        }
                    }
                }
                else if (nFlag == 1 && !gpRefernceValueReplace->isCIH())
                {
                    slot = gpAptEmptyCIH;
                }
                else
                {
                    slot = gpRefernceValueReplace;
                    gpRefernceValueReplace->AddRef();
                    --pnRefCount;
                }
            }
        }
        else
        {
            if (gpRefernceValueReplace == 0)
            {
                slot = gpUndefinedValue;
            }
            else
            {
                slot = gpRefernceValueReplace;
                gpRefernceValueReplace->AddRef();
            }
        }

        if (slot != pOld)
            pOld->Release();
    }
}

// ---------------------------------------------------------------------
// ReplaceReferences @0x82AE4DF0 -- the remap driver: stage {old, new, count},
// swap the registration callback for the replace form, re-register the directors
// + globals, then drive RegisterReferences (console AptValue vtbl slot 13) over
// the live values -- the snapshot table when the caller supplies one
// (CleanRemList), else the whole GC pool -- until the old value's references
// drain. Finally the replacement inherits the retargeted count and the mark
// callback is restored.
// ---------------------------------------------------------------------
void ReplaceReferences(AptValue* pOld, AptValue* pNew, AptValue** ppTable, int nCount)
{
    gpRefernceValue        = pOld;                           // dword_8324E554
    const u32 lnOldRefs = pOld->getRefCount();               // console (v+4 >> 14) & 0xFFF
    gpRefernceValueReplace = pNew;                           // off_8324E558
    pnRefCount             = static_cast<int>(lnOldRefs);    // dword_8324E55C

    AptValue* lpWalk = gpGCPoolManager->GetFirstAptValue();   // before the branch on the mode, 0x82AE4E30

    // Swap in the replace callback (dword_8324E4E8), saving the mark form.
    AptValue::ReferenceRegistrationCb const lpSavedCb = AptValue::sReferenceRegistrationCb;
    AptValue::sReferenceRegistrationCb = &ReferenceReplaceCb;

    // The non-pool-resident holders first: the current director's own slots +
    // the process globals (every target's director + the class registry).
    GetTargetSim()->mpAnimationTarget->RemoveCIHReferences();   // *(off_8324E574 + 0x18)
    AptRegisterGlobalReferences();

    nTemp1 = 0;                                              // dword_8324E560
    nTemp2 = 0;                                              // dword_8324E564

    if (pOld->getRefCount() > 1u)                            // console (bits & 0x3FFC000) > 0x4000
    {
        if (snUseNewWay && ppTable != 0)
        {
            // Snapshot-table mode: visit only the captured live values.
            for (int liIndex = 0; liIndex < nCount; ++ppTable)
            {
                AptValue* const lpEntry = *ppTable;
                if (lpEntry != 0 && lpEntry->mValueBitfield.mbIsAllocated)   // v15[1] < 0
                {
                    lpEntry->RegisterReferences();           // vtbl[13] -> the swapped cb
                    ++nTemp2;
                    if (pOld->getRefCount() == 1u || pnRefCount == 0)
                        break;                               // drained
                }
                if (lpEntry == pOld)
                    *ppTable = 0;                      // scrub the snapshot's own entry
                ++liIndex;
            }
        }
        else
        {
            // Pool mode: walk every live value until the references drain.
            while (lpWalk != 0 && pnRefCount > 0)
            {
                lpWalk->RegisterReferences();
                lpWalk = gpGCPoolManager->GetNextAptValue(lpWalk);   // off_8324D834 (reloaded, as the asm does)
                ++nTemp1;
                if (pOld->getRefCount() == 1u)
                    break;
            }
        }
    }

    // The replacement inherits the retargeted references' count
    // (newCount = new - remaining + old).
    if (pNew != 0)
        pNew->setRefCount(pNew->getRefCount()
                          - static_cast<u32>(pnRefCount) + lnOldRefs);

    // Restore the mark callback + clear the staging state.
    AptValue::sReferenceRegistrationCb = lpSavedCb;
    gpRefernceValue        = 0;
    gpRefernceValueReplace = 0;
    pnRefCount             = 0;
}
