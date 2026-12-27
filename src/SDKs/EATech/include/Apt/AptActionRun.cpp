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
#include "SDKs/EATech/include/Apt/AptValue/AptGCReleaseVector.h"   // gpValuesToRelease / AptValueVector (runStream's exit flush)
#include "SDKs/EATech/include/Apt/AptCIH.h"   // AddRef/Release on the CIH

// Defined in AptGlobals.cpp (off_8324D814); built by AptInit's AptValueInitialize @0x82B02800.
extern AptValue* gpUndefinedValue;

// The per-stream context resolve key -- console unk_8324E6B8, the AS "super"
// key (X360 runStream @0x82ADD440: `getVariable(a1, a3, 0, &unk_8324E6B8, 1, 1, 0)`
// stored at ctx+0x10). ⚠ CORRECTED 2026-08-05: this was previously resolved as
// "this" (gpAptThisKey), which broke CallMethod's supercall identity test (it
// compares call receivers against this slot) -- see AptGlobals.cpp StringPool::saConstant[StringPool::KU_NAME_SUPER].


const unsigned char* AptActionInterpreter::runStream(
    const unsigned char* pStream, AptCIH* pCIH, int nLength, AptCharacterInst* pCharInst)
{
    if (nLength == -1)
        thisStack.push(pCIH);

    LocalContextT ctx;
    ctx.mpCIH                 = pCIH;
    ctx.mpProgramCounter      = pStream;
    ctx.mpPendingReleaseValue = 0;
    ctx.mpPendingReleaseEnd   = 0;
    ctx.mpScopeVariable       = getVariable(pCIH, 0, &StringPool::saConstant[StringPool::KU_NAME_SUPER], 1, 1, 0);
    ctx.mbStop                = false;
    ctx.mpCharacterInst       = pCharInst;

    int nOpcode = -1;
    const bool bFunction = nLength >= 0;
    const int nSavedBase = mnStackBase;
    const unsigned char* const pEnd = pStream + nLength;   // of a function's own stream only
    mnStackBase = mOperandStack.mnTop;

    while (!mpAbortValue)
    {
        // The end of a `with` block gives its object back.
        if (ctx.mpProgramCounter == ctx.mpPendingReleaseEnd && ctx.mpPendingReleaseEnd)
        {
            ctx.mpPendingReleaseValue->Release();
            ctx.mpPendingReleaseValue = 0;
            ctx.mpPendingReleaseEnd = 0;
        }

        // A function that ends without a return leaves `undefined`.
        if (ctx.mbStop)
        {
            if (nOpcode == 0 && bFunction)
                stackPush(gpUndefinedValue);
            break;
        }

        nOpcode = *ctx.mpProgramCounter++;
        if (ctx.mpProgramCounter > pEnd && bFunction)
        {
            stackPush(gpUndefinedValue);
            break;
        }

        sGlobalTable[nOpcode](this, &ctx);
    }

    if (mOperandStack.mnTop > mnStackBase)
    {
        if (bFunction)
            stackPop(mOperandStack.mnTop - mnStackBase - 1);   // all but the result
        else
            stackPop(mOperandStack.mnTop - mnStackBase);
    }
    mnStackBase = nSavedBase;

    if (nLength == -1)
        thisStack.pop();

    // The values waiting for release go once the stack is empty but for an `undefined` (0x82ADD62C..0x82ADD664).
    const int nStackSize = mOperandStack.mnTop;
    bool bIdle = false;
    if (nStackSize == 0 || (nStackSize == 1 && stackAt(0) == gpUndefinedValue))
        bIdle = true;
    if (bIdle && gpValuesToRelease->GetNumValues() != 0)
        gpValuesToRelease->ReleaseValues();

    return ctx.mpProgramCounter;
}
