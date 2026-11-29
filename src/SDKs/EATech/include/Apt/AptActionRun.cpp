// ===========================================================================
// EATech Apt -- AptActionInterpreter::runStream, the ActionScript execution loop.
//   DECOMPILED from the PS3 EXTERNAL ELF @0x81BD50 (cross-checked vs X360 ARTIST
//   @0x82ADD440, whose dispatch confirmed sGlobalTable @ vaddr 0x82F73068).
//
// Runs an action bytecode stream against a CIH scope:
//   * top-level run (nLength == -1): push the CIH onto the target/CIH stack;
//   * build the LocalContextT (PC + CIH + scope + character instance);
//   * reserve a fresh operand-stack base (mnStackBase = current top) so the run's
//     temporaries can be unwound cleanly;
//   * DISPATCH LOOP: until a stop op (ctx.mbStop), the stream end (bounded mode),
//     or an abort (mnAbortValue): read the opcode byte, advance the PC, then call
//     sGlobalTable[opcode](this, &ctx); between ops, drop the pending temp once the
//     PC reaches its release marker;
//   * running off the end of a bounded stream pushes `undefined` as the result;
//   * UNWIND: release the operands left above the run's base -- all of them for a
//     top-level run, all-but-one for a bounded sub-stream (which returns its top
//     value); then restore the saved base and (top-level) pop the CIH stack.
// Returns the final program counter.
//
// x64: the PC is a real 64-bit pointer into the loaded action stream; nLength is a
// byte count, so `pStream + nLength` (the end) and the operand indexing are
// pointer-width-correct without a transcode.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"
#include "SDKs/EATech/include/Apt/AptString/StringPool.h"
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"
#include "SDKs/EATech/include/Apt/AptCIH.h"   // AddRef/Release on the CIH

// Defined in AptGlobals.cpp (off_8324D814); built by AptInit's AptValueInitialize @0x82B02800.
extern AptValue* gpUndefinedValue;

// The per-stream context resolve key -- console unk_8324E6B8, the AS "super"
// key (X360 runStream @0x82ADD440: `getVariable(a1, a3, 0, &unk_8324E6B8, 1, 1, 0)`
// stored at ctx+0x10). ⚠ CORRECTED 2026-08-05: this was previously resolved as
// "this" (gpAptThisKey), which broke CallMethod's supercall identity test (it
// compares call receivers against this slot) -- see AptGlobals.cpp StringPool::saConstant[StringPool::KU_NAME_SUPER].

// The GC deferred-release drain (gValuesToRelease.ReleaseValues), homed in
// AptGC.cpp; runStream's exit flush calls it under the console's stack-empty gate.
extern void AptFlushDeferredReleases();

const unsigned char* AptActionInterpreter::runStream(
    const unsigned char* pStream, AptCIH* pCIH, int nLength, AptCharacterInst* pCharInst)
{
    const bool bTopLevel = (nLength == -1);

    // Top-level run: push the running CIH onto the target/CIH stack.
    // (The entry top is snapshotted so the exit pop releases EXACTLY the pushed CIH
    // and restores the entry depth -- observably identical to the console's push/pop
    // when the nested handlers stay balanced, and it self-heals when an
    // un-homed nested path drifts the top; see the exit pop.)
    const int nSavedCIHTop = thisStack.mnTop;
    if (bTopLevel)
    {
        thisStack.mppItems[thisStack.mnTop] = pCIH;
        ++thisStack.mnTop;
        pCIH->AddRef();
    }

    // The per-run execution context.
    LocalContextT ctx;
    ctx.mpProgramCounter      = pStream;
    ctx.mpPendingReleaseValue = 0;
    ctx.mpPendingReleaseEnd = 0;
    ctx.mpCIH                 = pCIH;
    ctx.mpScopeVariable       = getVariable(pCIH, 0, &StringPool::saConstant[StringPool::KU_NAME_SUPER], 1, 1, 0);  // console: the "super" resolve @ctx+0x10
    ctx.mbStop                = false;
    ctx.mpCharacterInst       = pCharInst;

    // Reserve a fresh operand-stack base for this run (nested runs save/restore it).
    const int  nSavedBase = mnStackBase;
    const bool bRun       = (mpAbortValue == 0);
    mnStackBase = mOperandStack.mnTop;

    bool bRanOffEnd = false;
    int  nLastOpcode = -1;   // console v12 (r30, init -1): the last DISPATCHED opcode
    if (bRun)
    {
        const unsigned char* const pEnd = pStream + nLength;  // only meaningful when bounded
        while (true)
        {
            // Drop the pending temporary once the PC reaches its release marker.
            // (Null-guarded: a handler on a not-yet-complete x64 path can set the PC
            // marker with no value; the console always pairs them. FLAG hardening.)
            if (ctx.mpPendingReleaseEnd && ctx.mpProgramCounter == ctx.mpPendingReleaseEnd)
            {
                ctx.mpPendingReleaseValue->Release();
                ctx.mpPendingReleaseValue = 0;
                ctx.mpPendingReleaseEnd = 0;
            }
            if (ctx.mbStop)
                break;

            const unsigned char opcode = *ctx.mpProgramCounter;
            ++ctx.mpProgramCounter;
            nLastOpcode = opcode;

            // Bounded run that has walked past its end -> result is `undefined`.
            if (!bTopLevel && ctx.mpProgramCounter > pEnd)
            {
                bRanOffEnd = true;
                break;
            }

            sGlobalTable[opcode](this, &ctx);

            if (mpAbortValue)
                break;
        }
    }

    // The bounded-run RESULT INVARIANT (X360 @0x82ADD440 LABEL_14, `if (!v12 && v16)`):
    // a bounded run that stopped on the 0x00 terminator -- i.e. a function body that
    // fell off its end with NO explicit return value -- pushes the `undefined`
    // singleton as its result, exactly like the ran-past-the-end exit. Every caller
    // (CallMethodPop's unconditional result pop, the class-binding constructor pop,
    // ExecuteScriptFunction's result read) relies on one result per call; without
    // this push a void AS function made each of them consume an ENCLOSING operand
    // (the SendAptEvent undefined-name cascade). The abort exit skips it (LABEL_15).
    if (bRanOffEnd || (bRun && !mpAbortValue && !bTopLevel && nLastOpcode == 0))
    {
        mOperandStack.mppItems[mOperandStack.mnTop] = gpUndefinedValue;
        ++mOperandStack.mnTop;
        gpUndefinedValue->AddRef();
    }

    // Unwind the operands left above the run's base. A top-level (unbounded) run
    // releases all of them; a bounded sub-stream leaves its top value as the result.
    const int nFloor = bTopLevel ? mnStackBase : (mnStackBase + 1);
    while (mOperandStack.mnTop > nFloor)
    {
        // Null-guarded: the console never leaves a raw null on the operand stack
        // (its miss paths push the `undefined` singleton), but a not-yet-complete
        // x64 handler path can (e.g. a raw getVariable-result push) -- skip it
        // rather than AV in Release. FLAG hardening; observably identical on
        // valid streams.
        if (mOperandStack.mppItems[mOperandStack.mnTop - 1])
            mOperandStack.mppItems[mOperandStack.mnTop - 1]->Release();
        --mOperandStack.mnTop;
    }

    mnStackBase = nSavedBase;

    // Top-level run: pop the CIH off the target stack. Release the exact CIH this
    // run pushed (pCIH) and restore the entry depth rather than dereferencing an
    // unwritten slot on a drifted top (the 0xbaadf00d AV this replaces -- see the
    // entry note).
    if (bTopLevel)
    {
        pCIH->Release();
        thisStack.mnTop = nSavedCIHTop;
    }

    // The console exit flush (@0x82ADD440 tail): drain the GC deferred-release
    // vector when the operand stack is empty or holds only the undefined result
    // (`!*a1 || *a1 == 1 && *a1[2] == off_8324D814`, then the count-guarded
    // ReleaseValues(off_8324E51C)). AptFlushDeferredReleases (AptGC.cpp, over the
    // real gValuesToRelease) is empty-vector safe, subsuming the count guard.
    if (mOperandStack.mnTop == 0 || (mOperandStack.mnTop == 1 && mOperandStack.mppItems[0] == gpUndefinedValue))
        AptFlushDeferredReleases();

    return ctx.mpProgramCounter;
}
